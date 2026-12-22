<script setup lang="ts">
import grid from '../../screenshots/nam.png'
</script>

<template>
  <figure class="home-shot">
    <a :href="grid" aria-label="View the Ambient pedalboard example rig screenshot at full size">
      <img :src="grid" width="1080" height="720" fetchpriority="high" alt="NAM Grid with the Ambient pedalboard example rig and its NAM capture selected" />
    </a>
    <figcaption>An example rig with a NAM capture selected. Select the screenshot to view it at full size.</figcaption>
  </figure>
</template>
